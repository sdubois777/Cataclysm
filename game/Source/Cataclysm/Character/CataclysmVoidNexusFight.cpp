// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidNexusFight.h"

#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmNexusSeal.h"

int32 FCataclysmVoidNexusFight::ErasesDueBy(float Seconds)
{
	if (Seconds < 0.0f)
	{
		return 0;
	}
	const int32 Rounds = FMath::FloorToInt(Seconds / RoundSeconds);
	const float Into = Seconds - Rounds * RoundSeconds;
	const int32 ThisRound = Into < FirstEraseSeconds
		? 0
		: FMath::Min(ErasesInARound, 1 + FMath::FloorToInt((Into - FirstEraseSeconds) / SecondsBetweenErases));
	return Rounds * ErasesInARound + ThisRound;
}

TArray<FVector> FCataclysmVoidNexusFight::EraseFacings(const FVector& Facing, bool bTwo)
{
	return bTwo ? TArray<FVector>{Facing, -Facing} : TArray<FVector>{Facing};
}

double FCataclysmVoidNexusFight::WedgeReachesASealDegrees()
{
	// THE WEDGE'S EDGE IS A LINE FROM THE MIDDLE OF THE ROOM, and it touches a disc round the seal's middle at the angle
	// whose sine is the disc's radius over the seal's distance.
	const double Disc = ACataclysmNexusSeal::RadiusCm + ACataclysmPlayerCharacter::CapsuleRadiusCm();
	return EraseAngleDegrees / 2.0
		+ FMath::RadiansToDegrees(FMath::Asin(Disc / ACataclysmDungeonFloor::NexusSealFromMiddleCm));
}

double FCataclysmVoidNexusFight::TurnToLeaveASealClear(double Aimed, bool bTwo, const TArray<double>& Clear)
{
	const double Reaches = WedgeReachesASealDegrees();
	double Fewest = 0.0;
	for (const double Seal : Clear)
	{
		// HOW FAR OFF THE SEAL IT POINTS, and of two wedges, which lie on one line, the nearer.
		double Off = FMath::UnwindDegrees(Aimed - Seal);
		if (bTwo && FMath::Abs(Off) > 90.0)
		{
			Off -= FMath::Sign(Off) * 180.0;
		}
		if (FMath::Abs(Off) >= Reaches)
		{
			return 0.0;
		}
		// A TENTH OF A DEGREE PAST IT, so that rounding never says that the wedge laid there reaches the seal.
		const double Turn = (Off < 0.0 ? -1.0 : 1.0) * (Reaches + 0.1 - FMath::Abs(Off));
		if (Fewest == 0.0 || FMath::Abs(Turn) < FMath::Abs(Fewest))
		{
			Fewest = Turn;
		}
	}
	return Fewest;
}

// IT HOLDS BACK BY ITS LONGEST WARNING, so none of its own runs into the seals'.
static_assert(FCataclysmVoidNexusFight::RoundSmashWarningSeconds >= FCataclysmVoidNexusFight::SmashWarningSeconds
				  && FCataclysmVoidNexusFight::RoundSmashWarningSeconds >= FCataclysmVoidNexusFight::ShotWarningSeconds
				  && FCataclysmVoidNexusFight::RoundSmashWarningSeconds >= FCataclysmVoidNexusFight::EraseWarningSeconds,
	"The round Smash's is no longer its longest warning: `DevourAt` holds back by it.");

FCataclysmVoidNexusFight::EDevour FCataclysmVoidNexusFight::DevourAt(float Seconds)
{
	if (Seconds < 0.0f)
	{
		return EDevour::None;
	}
	const float Left = SecondsToDevour(Seconds);
	if (Left <= DevourDragSeconds)
	{
		return EDevour::Drag;
	}
	if (Left <= DevourDragSeconds + DevourWarningSeconds)
	{
		return EDevour::Flash;
	}
	if (Left <= DevourDragSeconds + DevourWarningSeconds + RoundSmashWarningSeconds)
	{
		return EDevour::Held;
	}
	return DevoursBy(Seconds) > 0 && Left > RoundSeconds - DevourRestSeconds ? EDevour::Rest : EDevour::None;
}

float FCataclysmVoidNexusFight::ResumeAt(float Seconds)
{
	const EDevour Now = DevourAt(Seconds);
	return Now == EDevour::None || Now == EDevour::Rest
		? Seconds
		: (DevoursBy(Seconds) + 1) * RoundSeconds - DevourDragSeconds - DevourWarningSeconds - RoundSmashWarningSeconds;
}

FVector FCataclysmVoidNexusFight::WayTo(const FVector& From, const FVector& To, const FVector& Fallback)
{
	const FVector Way = (To - From).GetSafeNormal2D();
	return Way.IsNearlyZero() ? Fallback.GetSafeNormal2D() : Way;
}
