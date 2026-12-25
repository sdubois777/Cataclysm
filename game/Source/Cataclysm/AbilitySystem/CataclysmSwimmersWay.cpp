// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSwimmersWay.h"

namespace CataclysmSwimmersWayFile
{
	/** So far apart the places of the head are kept. */
	constexpr double GrainCm = 8.0;
	constexpr double LongestStep = 1.0 / 60.0;
	/** The share of its length behind the snout where it is thickest. */
	constexpr float Thickest = 0.42f;

	/** A number from 0 to 1 that is always the same for the same one. */
	double Lot(double Number)
	{
		return FMath::Frac(FMath::Sin(Number * 12.9898 + 4.1) * 43758.5453);
	}

	double Nears(double Seconds, double Within)
	{
		return 1.0 - FMath::Exp(-Seconds / Within);
	}
}

FCataclysmSwimmersWay::FCataclysmSwimmersWay(float InLongCm, float InOwn, const FVector2D& Carrier)
	: Long(InLongCm), Own(InOwn), NearCm(InLongCm > 400.0f ? 150.0f : 80.0f), FarCm(InLongCm > 400.0f ? 340.0f : 200.0f), Was(Carrier)
{
	using namespace CataclysmSwimmersWayFile;
	Side = Lot(Own) > 0.5 ? 1.0 : -1.0;
	Faces = Own * UE_DOUBLE_TWO_PI;
	const FVector2D Ahead(FMath::Cos(Faces), FMath::Sin(Faces));
	// IT COMES FROM BEHIND AND PASSES ONCE BENEATH.
	Head = Carrier - Ahead * 120.0;
	for (int32 Index = 0; Index < FMath::CeilToInt32(Long / GrainCm) + 3; ++Index)
	{
		Trail.Add(Head - Ahead * Index * GrainCm);
	}
	ChooseAWay();
	bThrough = true;
	WayEndsAt = 1.6;
}

void FCataclysmSwimmersWay::ChooseAWay()
{
	using namespace CataclysmSwimmersWayFile;
	++WayNumber;
	bThrough = Lot(Own + WayNumber * 1.7) < 0.28;
	WantsCm = FMath::Lerp(NearCm, FarCm, Lot(Own + WayNumber * 3.1));
	WayEndsAt = Time + (bThrough ? 1.6 : 2.2 + 2.5 * Lot(Own + WayNumber * 5.3));
	if (bThrough && Lot(WayNumber * 2.3 + Own) > 0.5)
	{
		Side = -Side;
	}
}

void FCataclysmSwimmersWay::Go(const FVector2D& Carrier, float Seconds)
{
	const int32 Steps = FMath::Clamp(FMath::CeilToInt32(Seconds / CataclysmSwimmersWayFile::LongestStep - 0.01), 1, 12);
	const FVector2D From = Was;
	for (int32 Index = 1; Seconds > UE_SMALL_NUMBER && Index <= Steps; ++Index)
	{
		Step(FMath::Lerp(From, Carrier, static_cast<double>(Index) / Steps), Seconds / Steps);
	}
}

void FCataclysmSwimmersWay::Step(const FVector2D& Carrier, float Seconds)
{
	using namespace CataclysmSwimmersWayFile;
	Time += Seconds;
	CarrierGoes = FMath::Lerp(CarrierGoes, (Carrier - Was) / Seconds, Nears(Seconds, 0.10));
	Was = Carrier;
	const double Runs = CarrierGoes.Size();
	if (Time > WayEndsAt)
	{
		ChooseAWay();
	}

	// AHEAD OF A RUNNER, so that the middle of the body stays by it.
	const FVector2D Middle = Carrier + CarrierGoes.GetSafeNormal() * FMath::Min(Runs * 0.42, 0.42 * Long);
	const double Off = FMath::Max((Head - Middle).Size(), 1.0);
	const FVector2D Out = (Head - Middle) / Off;
	const FVector2D Round = FVector2D(-Out.Y, Out.X) * Side;
	bThrough = bThrough && Off > 60.0;
	FVector2D Wants;
	if (bThrough)
	{
		Wants = Round * 0.25 - Out;
	}
	else
	{
		// NARROWER ROUND ONE THAT RUNS.
		const double Ring = WantsCm * (1.0 - 0.45 * FMath::Min(Runs / 600.0, 1.0));
		Wants = Round + Out * FMath::Clamp((Ring - Off) / 90.0, -1.2, 1.2);
	}
	// FARTHER BEHIND, FASTER.
	const double Beside = StillCmPerSecond * (1.0 + 0.25 * FMath::Sin(Time * 0.9 + Own * 6.0)) + FMath::Max(0.0, Off - FarCm) * 1.6;
	const FVector2D Goes = CarrierGoes + Wants.GetSafeNormal() * Beside;
	const double Turn = FMath::FindDeltaAngleRadians(Faces, FMath::Atan2(Goes.Y, Goes.X));
	// SLOWER WHILE IT TURNS ROUND, as anything that swims.
	const double Fast = FMath::Max(Goes.Size() * (0.3 + 0.7 * FMath::Max(0.0, FMath::Cos(Turn))), 0.6 * StillCmPerSecond);
	Speed = FMath::Lerp(Speed, Fast, Nears(Seconds, 0.12));
	const double Most = Speed / (Long > 400.0f ? 95.0 : 55.0) * Seconds;
	Faces += FMath::Clamp(Turn * Nears(Seconds, 0.18), -Most, Most);
	Head += FVector2D(FMath::Cos(Faces), FMath::Sin(Faces)) * Speed * Seconds;
	Beat += Seconds * (2.4 + Speed / 140.0);

	if ((Head - Trail[0]).Size() >= GrainCm)
	{
		Trail.Insert(Head, 0);
	}
	double Kept = 0.0;
	int32 Last = 0;
	while (Last + 1 < Trail.Num() && Kept < Long * 1.05)
	{
		Kept += (Trail[Last] - Trail[Last + 1]).Size();
		++Last;
	}
	Trail.SetNum(Last + 1, EAllowShrinking::No);

	const FVector2D From = At(Thickest) - Carrier;
	const double Away = From.Size();
	if (Away > NeverFartherCm)
	{
		const FVector2D Back = From / Away * (Away - NeverFartherCm);
		Head -= Back;
		for (FVector2D& Place : Trail)
		{
			Place -= Back;
		}
	}
}

FVector2D FCataclysmSwimmersWay::At(float Share) const
{
	double Left = Share * Long;
	FVector2D From = Head;
	for (const FVector2D& Next : Trail)
	{
		const double Between = (Next - From).Size();
		if (Between >= Left && Between > 0.0)
		{
			return FMath::Lerp(From, Next, Left / Between);
		}
		Left -= Between;
		From = Next;
	}
	return From;
}

void FCataclysmSwimmersWay::Back(FVector2D (&Out)[Places]) const
{
	FVector2D Plain[Places];
	for (int32 Index = 0; Index < Places; ++Index)
	{
		Plain[Index] = At(static_cast<float>(Index) / (Places - 1));
	}
	for (int32 Index = 0; Index < Places; ++Index)
	{
		const double Share = static_cast<double>(Index) / (Places - 1);
		const FVector2D Along = (Plain[FMath::Max(Index - 1, 0)] - Plain[FMath::Min(Index + 1, Places - 1)]).GetSafeNormal();
		// THE TAIL SWINGS WIDER THAN THE HEAD, and the swing runs down the body.
		const double Swings = FMath::Sin(Beat - Share * 7.5) * 0.055 * Long * (0.25 + 0.9 * Share * Share);
		Out[Index] = Plain[Index] + FVector2D(-Along.Y, Along.X) * Swings;
	}
}
