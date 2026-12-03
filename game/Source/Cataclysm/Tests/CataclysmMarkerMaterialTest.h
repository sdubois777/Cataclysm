// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Materials/MaterialInstanceDynamic.h"

/**
 * What a mesh drawn with `/Game/Effects/M_TelegraphMarker` shows, read from its material instance. Shared by the tests
 * that check a mesh drawn with that material is visible once the world clock runs: the Demonic Guide's prints, ring and
 * tether (`CataclysmDungeonModifierEffectsTests.cpp`) and the remains disc (`CataclysmRemainsTests.cpp`). Moved here from
 * the first of those on 2026-12-03, when the second needed it.
 */
namespace CataclysmMarkerMaterialTest
{
	/**
	 * How much of its opacity a mesh drawn with `/Game/Effects/M_TelegraphMarker` shows at `Local`, a point in the
	 * mesh's own space, when the world clock reads `WorldSeconds`: `Opacity` times the material's sweep mask, or -1 when
	 * a parameter cannot be read. Each parameter resolves through the parent material when the instance does not set
	 * it, so a parameter left alone is read at the material's own default.
	 *
	 * THE MASK AS `tools/generate_telegraph_material.py` BUILDS IT, term for term (`sweep_mask`):
	 *     Progress = saturate((Time - SweepStartTime) / max(SweepDuration, 0.0001))
	 *     Where    = length((LocalPosition - SweepOrigin) * SweepScale)
	 *     inside   = 1 - ceil(saturate(Where - Progress))
	 *     after    = 1 - ceil(saturate((Progress - SweepBand) - Where))
	 * `tools/tests/test_marker_material_draws_what_it_is_told.py` holds the generator to the same terms.
	 */
	inline float MarkerMaterialShows(const UMaterialInstanceDynamic* Paint, const FVector& Local, double WorldSeconds)
	{
		if (!Paint)
		{
			return -1.0f;
		}
		float Opacity = 0.0f;
		float Start = 0.0f;
		float Duration = 0.0f;
		float Band = 0.0f;
		FLinearColor Origin;
		FLinearColor Scale;
		if (!Paint->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Opacity")), Opacity)
			|| !Paint->GetScalarParameterValue(FMaterialParameterInfo(TEXT("SweepStartTime")), Start)
			|| !Paint->GetScalarParameterValue(FMaterialParameterInfo(TEXT("SweepDuration")), Duration)
			|| !Paint->GetScalarParameterValue(FMaterialParameterInfo(TEXT("SweepBand")), Band)
			|| !Paint->GetVectorParameterValue(FMaterialParameterInfo(TEXT("SweepOrigin")), Origin)
			|| !Paint->GetVectorParameterValue(FMaterialParameterInfo(TEXT("SweepScale")), Scale))
		{
			return -1.0f;
		}
		const double Progress = FMath::Clamp((WorldSeconds - Start) / FMath::Max<double>(Duration, 0.0001), 0.0, 1.0);
		const double Where = ((Local - FVector(Origin.R, Origin.G, Origin.B)) * FVector(Scale.R, Scale.G, Scale.B)).Size();
		const double Inside = 1.0 - FMath::CeilToDouble(FMath::Clamp(Where - Progress, 0.0, 1.0));
		const double After = 1.0 - FMath::CeilToDouble(FMath::Clamp((Progress - Band) - Where, 0.0, 1.0));
		return static_cast<float>(Opacity * Inside * After);
	}

	/** The clock the checks read the material at: well into a floor, as the game's is. */
	constexpr double WellIntoAFloorSeconds = 100.0;
}
