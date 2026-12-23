// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * The area one strike reaches: where its middle is and how far it reaches from there. The Singularity's tree, stage 2
 * (2026-12-21), for Toward the Middle's "enemies in the inner half of an area you strike".
 *
 * THE CENTRE IS WHERE THE STRIKE LANDS, and the player for a sweep round or in front of them, the basic attack in melee
 * included: the owner's page of 2026-12-21, "What the words mean". A strike at two ends at once -- a blink's, where it left
 * and where it arrived -- has two, and an enemy is measured from the nearer.
 *
 * SET BY THE PLACES THAT STRIKE A CIRCLE OR A SWEEP (`UCataclysmSkillTemplate::StrikingArea`, a projectile's burst), and
 * unset for a blow that reaches no area: a shot's contact, a line, a charge's path, an aura's pulse, and a placed
 * circle that can take one enemy only.
 */
struct FCataclysmStruckArea
{
	TArray<FVector, TInlineAllocator<2>> Centres;
	float RadiusCm = 0.0f;

	FCataclysmStruckArea() = default;
	FCataclysmStruckArea(const FVector& Centre, float InRadiusCm) : RadiusCm(InRadiusCm) { Centres.Add(Centre); }
	FCataclysmStruckArea(const FVector& One, const FVector& Other, float InRadiusCm) : RadiusCm(InRadiusCm)
	{
		Centres.Add(One);
		Centres.Add(Other);
	}

	/** How far from the middle a place lies, along the floor: 0 in the middle, 1 at the edge and past it. */
	float ShareOfTheWayToTheEdge(const FVector& Place) const
	{
		if (RadiusCm <= 0.0f || Centres.IsEmpty())
		{
			return 1.0f;
		}
		double Nearest = TNumericLimits<double>::Max();
		for (const FVector& Centre : Centres)
		{
			Nearest = FMath::Min(Nearest, FVector::Dist2D(Centre, Place));
		}
		return static_cast<float>(FMath::Clamp(Nearest / RadiusCm, 0.0, 1.0));
	}

	/** Whether a place lies in the inner half: at most half the reach from the middle. */
	bool InnerHalfHolds(const FVector& Place) const { return ShareOfTheWayToTheEdge(Place) <= 0.5f; }
};
