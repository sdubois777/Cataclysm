// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmSiegeMotion.h"
#include "Dungeon/CataclysmSiege.h"

const FVector FCataclysmSiegePose::WallFoot(-162.0, 0.0, 0.0);
const FVector FCataclysmSiegePose::CatapultAxle(50.0, 0.0, 60.0);
const FVector FCataclysmSiegePose::CatapultStone(-232.0, 0.0, 147.0);
const FVector FCataclysmSiegePose::TrebuchetAxle(97.0, 0.0, 639.0);
const FVector FCataclysmSiegePose::TrebuchetHangs(222.1, 0.0, 762.8);
const FVector FCataclysmSiegePose::TrebuchetTip(-459.0, 0.0, 89.0);

namespace
{
	/** The catapult's arm meets the pad of its beam, and the trebuchet's stands upright. */
	constexpr double CatapultStrikesAt = 74.4;
	constexpr double TrebuchetStandsAt = 134.7;
	constexpr double SlingLies = -2.0;
	constexpr double SlingOpens = -290.0;

	double Smoothly(double Share)
	{
		const double At = FMath::Clamp(Share, 0.0, 1.0);
		return At * At * (3.0 - 2.0 * At);
	}
}

float FCataclysmSiegePose::BeginsBefore(ECataclysmSiegeWeapon Weapon)
{
	return Weapon == ECataclysmSiegeWeapon::Trebuchet ? 0.6f : Weapon == ECataclysmSiegeWeapon::Catapult ? 0.14f : 0.0f;
}

FCataclysmSiegePose FCataclysmSiegePose::At(ECataclysmSiegeWeapon Weapon, double T)
{
	FCataclysmSiegePose Pose;
	Pose.SlingPitch = SlingLies;
	const double Before = BeginsBefore(Weapon);
	if (T <= -Before || T >= OverAfterSeconds)
	{
		return Pose;
	}
	const double Stroke = Before > 0.0 ? FMath::Clamp((T + Before) / Before, 0.0, 1.0) : 1.0;
	switch (Weapon)
	{
	case ECataclysmSiegeWeapon::Bombard:
	{
		// BACK IN THREE FRAMES, and slowly to where it stood.
		const double Back = FMath::Min(T / 0.05, 1.0) * (1.0 - Smoothly((T - 0.35) / 1.5));
		Pose.KickCm = 40.0 * Back;
		Pose.WallCm = 14.0 * Back;
		Pose.WallPitch = 5.0 * Back;
		Pose.KickPitch = 2.4 * FMath::Exp(-5.0 * T) * FMath::Abs(FMath::Sin(11.0 * T + 0.5));
		Pose.bLoaded = false;
		break;
	}
	case ECataclysmSiegeWeapon::Catapult:
	{
		const double Quivers = T > 0.0 ? 10.0 * FMath::Exp(-4.0 * T) * FMath::Abs(FMath::Sin(13.0 * T)) : 0.0;
		const double Wound = Smoothly((T - 1.8) / 4.6);
		Pose.ArmPitch = -(CatapultStrikesAt * Stroke * Stroke - Quivers) * (1.0 - Wound);
		Pose.KickPitch = T > 0.0 ? 1.3 * FMath::Exp(-6.0 * T) * FMath::Sin(25.0 * T) : 0.0;
		Pose.bLoaded = T < 0.0 || T > 6.8;
		Pose.bHooked = T > 6.4;
		break;
	}
	default:
	{
		const double After = FMath::Max(T, 0.0);
		const double Wound = Smoothly((After - 4.0) / 4.8);
		Pose.ArmPitch = -(TrebuchetStandsAt * FMath::Pow(Stroke, 1.8) + 34.0 * FMath::Exp(-0.9 * After) * FMath::Sin(3.2 * After)) * (1.0 - Wound);
		Pose.WeightPitch = 18.0 * (T < 0.0 ? Stroke * Stroke : FMath::Exp(-0.7 * After) * FMath::Cos(2.9 * After)) * (1.0 - Wound);
		const double Hangs = SlingOpens - 160.0 * (1.0 - FMath::Exp(-3.0 * After));
		// ONCE IT HANGS, straight down is straight down however often it has gone round.
		Pose.SlingPitch = T < 0.0 ? SlingLies + (SlingOpens - SlingLies) * FMath::Pow(Stroke, 2.2) : FMath::Lerp(After > 4.0 ? Hangs + 360.0 : Hangs, SlingLies, Wound);
		Pose.bLoaded = T < 0.0 || T > 9.0;
		break;
	}
	}
	return Pose;
}

FVector FCataclysmSiegePose::Turned(const FVector& Axle, double Pitch, const FVector& Place)
{
	return Axle + FRotator(Pitch, 0.0, 0.0).RotateVector(Place - Axle);
}

FVector FCataclysmSiegePose::Leaves(ECataclysmSiegeWeapon Weapon)
{
	switch (Weapon)
	{
	case ECataclysmSiegeWeapon::Bombard:
		return FVector(278.0, 0.0, 93.0);
	case ECataclysmSiegeWeapon::Catapult:
		return Turned(CatapultAxle, -CatapultStrikesAt, CatapultStone);
	default:
		return Turned(TrebuchetAxle, -TrebuchetStandsAt, TrebuchetTip) + FRotator(SlingOpens, 0.0, 0.0).RotateVector(FVector(SlingCm, 0.0, 0.0));
	}
}
